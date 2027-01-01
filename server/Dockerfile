# Build this from the root of the repository, because the mock stick has the page and the screen of the firmware.
FROM node:24-alpine AS build
WORKDIR /app/server
COPY server/package.json server/package-lock.json ./
RUN npm ci
COPY firmware/CHANGELOG.md ../firmware/
COPY firmware/components ../firmware/components
COPY server ./
RUN npm run build

FROM node:24-alpine
ENV NODE_ENV=production NETSTICK_DATA=/data NETSTICK_DOCKER=1
WORKDIR /app
COPY server/package.json server/package-lock.json ./
RUN npm ci --omit=dev && npm cache clean --force
COPY LICENSE THIRD-PARTY-NOTICES.md ./
COPY server/src ./src
COPY --from=build /app/server/dist ./dist
COPY --from=build /app/server/dist-mock/mock-stick.mjs ./dist-mock/
RUN mkdir /data && chown node:node /data
USER node
VOLUME /data
EXPOSE 7842 7843
HEALTHCHECK --interval=30s --timeout=5s --start-period=10s \
  CMD node -e "fetch('http://127.0.0.1:'+(process.env.NETSTICK_PORT||7842)+'/api/health').then(r=>process.exit(r.ok?0:1),()=>process.exit(1))"
CMD ["node", "--disable-warning=ExperimentalWarning", "src/main.ts"]
